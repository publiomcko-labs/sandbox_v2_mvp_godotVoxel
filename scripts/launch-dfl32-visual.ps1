param(
    [string]$ArtifactZip='',
    [string]$ArtifactRoot='',
    [switch]$PreflightOnly
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$contract=Get-Content -LiteralPath (Join-Path $root 'docs/V3_4_DFL_CONTRACT.json') -Raw | ConvertFrom-Json
$record=@($contract.results | Where-Object {$_.stage -eq 'DFL3'})
if($record.Count -ne 1) {throw 'Missing unique approved DFL3 record'}
if($record[0].dfl31.status -ne 'PASS') {throw 'Historical DFL3.2 baseline must remain approved'}
$approved=$record[0].dfl32
if($null -eq $approved -or $approved.status -ne 'PASS') {
    throw 'DFL3.2 not yet approved: launcher rejects an unvalidated build'
}
$candidate=[string]$approved.validated_commit
$run=[long]$approved.run_ids.native
$hash=[string]$approved.environment.native_sha256
if($candidate -notmatch '^[a-f0-9]{40}$' -or $run -lt 1 -or
   $hash -notmatch '^[a-fA-F0-9]{64}$') {throw 'Incomplete DFL3.2 pinned runtime'}
if($candidate -ne 'e93ef6676888047e3f335bff204c455add2bf54a' -or
   $run -ne 46408654644 -or
   $hash -ne '004CD41B5390242142A922D91DFBABE1BE6FC01BADD150F59123F04E6E5DDD52') {
    throw 'DFL3.2 launcher artifact pins do not match approved GPU runtime'
}
# A clean shallow checkout may not contain the immutable approved runtime
# commit. Fetch that exact object without changing branch or worktree.
& git -C $root cat-file -e "$candidate^{commit}" 2>$null
if($LASTEXITCODE -ne 0) {
    & git -C $root fetch --no-tags --no-recurse-submodules origin $candidate
    if($LASTEXITCODE -ne 0) { throw 'Cannot fetch pinned DFL3 runtime commit' }
}
& git -C $root diff --quiet $candidate HEAD -- native third_party.lock godot/scripts godot/scenes godot/mods
if($LASTEXITCODE -ne 0) { throw 'Source differs from approved DFL3 runtime' }
& git -C $root diff --quiet HEAD -- native third_party.lock godot/scripts godot/scenes godot/mods
if($LASTEXITCODE -ne 0) { throw 'Uncommitted runtime source changes' }
if((Get-Process -Id $PID).SessionId -eq 0) { throw 'Interactive desktop required' }
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count) { throw 'Concurrent Godot process' }
$runRoot=Join-Path $root ("reports/generated/dfl32-human-"+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
$stageDir=Join-Path $runRoot 'native'
New-Item -ItemType Directory -Force $stageDir | Out-Null
if($ArtifactZip -and $ArtifactRoot) { throw 'Use only one of -ArtifactZip or -ArtifactRoot' }
if($ArtifactRoot) {
    $stageDir=(Resolve-Path -LiteralPath $ArtifactRoot).Path
} elseif($ArtifactZip) {
    $ArtifactZip=(Resolve-Path -LiteralPath $ArtifactZip).Path
    Expand-Archive -LiteralPath $ArtifactZip -DestinationPath $stageDir
} elseif(Get-Command gh.exe -ErrorAction SilentlyContinue) {
    & gh.exe run download $run --repo 'publiomcko-labs/sandbox_v2_mvp_godotVoxel' --name 'v3-native-integration-evidence' --dir $stageDir
    if($LASTEXITCODE -ne 0) { throw 'Pinned DFL3.2 native run artifact unavailable' }
} else { throw 'GitHub CLI required or pass -ArtifactZip from validated native run' }
$dll='godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach($relative in @($dll,'extension_api.json')) {
    $src=Join-Path $stageDir $relative
    if(!(Test-Path -LiteralPath $src)) { throw "Missing approved native artifact: $relative" }
    $dest=Join-Path $root $relative
    New-Item -ItemType Directory -Force (Split-Path -Parent $dest) | Out-Null
    Copy-Item -LiteralPath $src -Destination $dest -Force
}
if((Get-FileHash -LiteralPath (Join-Path $root $dll) -Algorithm SHA256).Hash -ne $hash) {
    throw 'DFL3.2 native DLL SHA256 mismatch'
}
& (Join-Path $root 'scripts/bootstrap-windows.ps1') -RuntimeOnly
if(!$?) { throw 'Pinned Godot runtime unavailable' }
$godotHash=(Get-FileHash -LiteralPath (Join-Path $root '.tools/godot.exe') -Algorithm SHA256).Hash
if($godotHash -ne [string]$approved.environment.godot_sha256) {
    throw "Pinned DFL3.2 Godot executable SHA256 mismatch: $godotHash"
}
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    "res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
if($PreflightOnly) {
    Write-Host "DFL32_LAUNCHER_PREFLIGHT_PASS commit=$candidate native_run=$run dll_sha256=$hash godot_sha256=$godotHash"
    return
}
$env:V3_WORLD_ROOT=Join-Path $runRoot 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='dfl32_human'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
New-Item -ItemType Directory -Force $env:V3_WORLD_ROOT | Out-Null
$stdout=Join-Path $runRoot 'stdout.txt'
$stderr=Join-Path $runRoot 'stderr.txt'
$editor=Join-Path $root '.tools/godot.exe'
$project=Join-Path $root 'godot'
Write-Host "DFL32_VISUAL_START commit=$candidate native_run=$run"
Write-Host 'DFL3.2: use normal mouse-controlled 1.5m brushes, excavating the lake shore progressively.'
Write-Host 'The water activates only after physical SDF continuity below lake level, including repeated submerged strokes.'
Write-Host 'Press G to toggle the inlet and inspect upstream-to-downstream draining.'
Write-Host 'DFL3.2 is volatile until DFL5: moving water cannot be safely saved/reopened.'
$p=Start-Process -FilePath $editor -ArgumentList @('--path',('"'+$project+'"'),
    '--rendering-method','gl_compatibility','res://scenes/v3_dfl_flow_main.tscn') -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$null=$p.Handle
$p.WaitForExit()
$p.WaitForExit()
$meta=[ordered]@{
    commit=$candidate;native_run=$run;native_sha256=$hash;
    engine_sha256=(Get-FileHash -LiteralPath $editor -Algorithm SHA256).Hash
    exit_code=$p.ExitCode;quality='HUMAN_VISUAL_REVIEW_REQUIRED';
    persistence='BLOCKED_UNTIL_DFL5'
}
$meta | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'metadata.json') -Encoding UTF8
if(Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:') {
    throw "DFL3.2 human evaluation runtime error; logs=$runRoot"
}
if($p.ExitCode -ne 0) {
    Write-Warning 'DFL3 flow session ended without a clean checkpoint (expected until DFL5).'
}
Write-Host "DFL32_VISUAL_EVIDENCE=$runRoot"
