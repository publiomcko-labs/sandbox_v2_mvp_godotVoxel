param(
    [ValidateSet('lake','ocean')][string]$Spawn='lake',
    [string]$ArtifactZip=''
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$c=Get-Content -LiteralPath (Join-Path $root 'docs/V3_4_DFL_CONTRACT.json') -Raw | ConvertFrom-Json
$dfl1=@($c.stages | Where-Object { $_.id -eq 'DFL1' })[0]
if ($dfl1.status -ne 'PASS') { throw 'DFL1 gate is not approved in the checked-in contract' }
$results=@($c.results | Where-Object { $_.stage -eq 'DFL1' })
if ($results.Count -ne 1) { throw 'DFL1 validation record not uniquely pinned' }
$record=$results[0]
$candidate=[string]$record.validated_commit
$run=[long]$record.run_ids.native
$expectedDll=[string]$record.environment.native_sha256
if ($candidate -notmatch '^[a-f0-9]{40}$' -or $run -lt 1 -or
    $expectedDll -notmatch '^[a-fA-F0-9]{64}$') { throw 'Invalid pinned DFL1 candidate/runner/hash' }
& git -C $root diff --quiet $candidate HEAD -- godot native third_party.lock
if ($LASTEXITCODE -ne 0) { throw 'Runtime tree differs from DFL1 validated commit' }
& git -C $root diff --quiet HEAD -- godot native third_party.lock
if ($LASTEXITCODE -ne 0) { throw 'Uncommitted runtime modification detected' }
if ((Get-Process -Id $PID).SessionId -eq 0) { throw 'Interactive graphical desktop required' }
if (@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count -gt 0) { throw 'Close other Godot processes first' }
$stamp=[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff')
$runRoot=Join-Path $root "reports/generated/dfl1-visual-$stamp"
$stage=Join-Path $runRoot 'native'
New-Item -ItemType Directory -Force $stage | Out-Null
if ($ArtifactZip) {
    $ArtifactZip=(Resolve-Path -LiteralPath $ArtifactZip).Path
    Expand-Archive -LiteralPath $ArtifactZip -DestinationPath $stage
} elseif (Get-Command gh.exe -ErrorAction SilentlyContinue) {
    & gh.exe run download $run --repo 'publiomcko-labs/sandbox_v2_mvp_godotVoxel' --name 'v3-native-integration-evidence' --dir $stage
    if ($LASTEXITCODE -ne 0) { throw 'Approved native artifact unavailable' }
} else {
    throw 'GitHub CLI unavailable; supply -ArtifactZip with the pinned run artifact'
}
$dll='godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach ($p in @($dll,'extension_api.json')) {
    $src=Join-Path $stage $p
    if (!(Test-Path -LiteralPath $src)) { throw "Pinned artifact missing $p" }
    $dst=Join-Path $root $p
    New-Item -ItemType Directory -Force (Split-Path -Parent $dst) | Out-Null
    Copy-Item -LiteralPath $src -Destination $dst -Force
}
if ((Get-FileHash -LiteralPath (Join-Path $root $dll) -Algorithm SHA256).Hash -ne $expectedDll) {
    throw 'Native DFL1 DLL SHA256 mismatch'
}
& (Join-Path $root 'scripts/bootstrap-windows.ps1') -RuntimeOnly
if (!$?) { throw 'Pinned Godot runtime bootstrap failed' }
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    "res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $runRoot 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID="dfl1_visual_$Spawn"
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN=if ($Spawn -eq 'ocean') {'0,22,-230'} else {'0,22,18'}
New-Item -ItemType Directory -Force $env:V3_WORLD_ROOT | Out-Null
$stdout=Join-Path $runRoot 'stdout.txt'
$stderr=Join-Path $runRoot 'stderr.txt'
$editor=Join-Path $root '.tools/godot.exe'
$project=Join-Path $root 'godot'
Write-Host "DFL1_VISUAL_START candidate=$candidate native_run=$run spawn=$Spawn"
Write-Host 'Explore in free-flight: WASD E/Q, mouse; close window to flush and exit. DFL1 water is STATIC; no flow or swimming physics.'
$p=Start-Process -FilePath $editor -ArgumentList @('--path',('"'+$project+'"'),
    '--rendering-method','gl_compatibility','res://scenes/v3_dfl_main.tscn') -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$null=$p.Handle
$p.WaitForExit()
$p.WaitForExit()
$metadata=[ordered]@{
    commit=$candidate
    native_run=$run
    native_sha256=$expectedDll
    engine_sha256=(Get-FileHash -LiteralPath $editor -Algorithm SHA256).Hash
    spawn=$Spawn
    exit_code=$p.ExitCode
    quality='HUMAN_VISUAL_REVIEW_REQUIRED'
}
$metadata | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'metadata.json') -Encoding UTF8
if ($null -eq $p.ExitCode -or $p.ExitCode -ne 0 -or
    !(Select-String -LiteralPath $stdout -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS') -or
    (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:')) {
    throw "DFL1 visual run failed; logs=$runRoot"
}
Write-Host "DFL1_VISUAL_EXIT_PASS evidence=$runRoot"
