param(
    [string]$OutputRoot='reports/generated/dfl4',
    [ValidateSet('base','chain','annex','basin','legacy_annex')][string]$Scenario='base'
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project=Join-Path $root 'godot'
$godot=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $godot) -or !(Test-Path $dll)) {
    throw 'DFL4 needs new built native DLL and pinned Godot'
}
if((Get-Process -Id $PID).SessionId -eq 0) {
    throw 'DFL4 interactive Windows desktop required'
}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count) {
    throw 'Concurrent Godot process'
}
Add-Type -AssemblyName System.Windows.Forms
$bounds=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds
if($bounds.Width -lt 1920 -or $bounds.Height -lt 1080) {
    throw 'DFL4 requires GL Compatibility interactive 1920x1080'
}
if(![IO.Path]::IsPathRooted($OutputRoot)) {$OutputRoot=Join-Path $root $OutputRoot}
$dir=Join-Path $OutputRoot ("single-world-"+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $dir 'worlds') | Out-Null
$cache=Join-Path $project '.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    "res://sandbox_native.gdextension"+[Environment]::NewLine,
    (New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $dir 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='dfl4_integrated_1'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:DFL4_DOMAIN_MODE='1'
$env:DFL4_GAMEPLAY_CASE=$Scenario
$env:DFL4_OUTPUT=$dir
$env:DFL4_DIAGNOSTIC_ROOT=$dir
$env:DFL4_JSON=Join-Path $dir 'metadata.json'
$stdout=Join-Path $dir 'stdout.txt'
$stderr=Join-Path $dir 'stderr.txt'
Write-Host "DFL4_E2E_START runtime=$(& git -C $root rev-parse HEAD) out=$dir"
$p=Start-Process -FilePath $godot -ArgumentList @(
    '--path',('"'+$project+'"'),
    '--rendering-method','gl_compatibility',
    '--script','res://tests/dfl4_gameplay_harness.gd'
    ) -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$null=$p.Handle
# A GDScript coroutine error can abort _capture without quitting Godot.
# Detect that real failure within two seconds instead of waiting for the
# entire gameplay timeout and misreporting a hydraulic stall.
$maxTime=$(if($Scenario -eq 'chain'){350000}else{200000})
$deadline=(Get-Date).AddMilliseconds($maxTime)
$exited=$false
while((Get-Date) -lt $deadline) {
    if($p.WaitForExit(2000)) {
        $exited=$true
        break
    }
    if((Test-Path -LiteralPath $stderr) -and
       (Select-String -LiteralPath $stderr -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:' -Quiet)) {
        $p.Kill()
        $p.WaitForExit()
        throw "DFL4_GAMEPLAY_SCRIPT_FAILURE dir=$dir"
    }
}
if(!$exited) {
    $p.Kill();$p.WaitForExit()
    throw "DFL4_GAMEPLAY_TIMEOUT dir=$dir"
}
$p.WaitForExit()
Get-Content -LiteralPath $stdout | Select-Object -Last 14
Get-Content -LiteralPath $stderr | Select-Object -Last 14
if($p.ExitCode -ne 0 -or
    !(Test-Path $env:DFL4_JSON) -or
    !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL4_GAMEPLAY_PASS') -or
    (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:')) {
    throw "DFL4_GAMEPLAY_FAIL code=$($p.ExitCode) dir=$dir"
}
$meta=Get-Content -LiteralPath $env:DFL4_JSON -Raw|ConvertFrom-Json
if($meta.status -ne 'PASS' -or @($meta.screenshots).Count -lt 2 -or
   ($Scenario -eq 'chain' -and (
    !$meta.chain_requested -or
    $meta.chain_first_spill_litres -le 0 -or
    $meta.chain_second_spill_litres -le 0)) -or
   ($Scenario -eq 'legacy_annex' -and (
    !$meta.legacy_case_requested -or
    !$meta.legacy_distal_rock_confirmed -or
    $meta.legacy_distal_rock_samples -lt 18 -or
    $meta.sdf_verified_camera_views -lt 2)) -or
   ($Scenario -eq 'annex' -and (
    !$meta.annex_case_requested -or
    !$meta.annex_physical_proof -or
    $meta.annex_owner_litres -le 0 -or
    $meta.annex_owner_capacity_litres -le $meta.annex_owner_litres -or
    $meta.mesh_sdf_checked -lt 8 -or
    $meta.sdf_verified_camera_views -lt 2)) -or
   ($Scenario -eq 'basin' -and (
    !$meta.basin_case_requested -or
    !$meta.basin_physical_proof -or
    $meta.basin_owner_litres -lt 1000 -or
    $meta.basin_capacity_litres -le $meta.basin_owner_litres -or
    $meta.sdf_verified_camera_views -lt 2))) {
    throw "DFL4_GAMEPLAY_EVIDENCE_FAIL dir=$dir"
}
$build=[ordered]@{
    runtime_sha=(& git -C $root rev-parse HEAD).Trim()
    native_sha256=(Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    godot_sha256=(Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash
    renderer='GL Compatibility'
    viewport='1920x1080'
    stroke_radius_m=1.5
    single_world=$true
    scenario=$Scenario
    hydro_persistence='NOT_IMPLEMENTED until DFL5'
}
$build|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $dir 'build.json') -Encoding UTF8
Write-Host "DFL4_E2E_PASS $dir"
