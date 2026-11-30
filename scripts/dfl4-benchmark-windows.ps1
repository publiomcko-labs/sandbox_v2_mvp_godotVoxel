param(
    [string]$OutputRoot='reports/generated/dfl4-benchmark',
    [ValidateSet('normal','legacy')][string]$BrushMode='normal'
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project=Join-Path $root 'godot'
$godot=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $godot) -or !(Test-Path $dll)) {throw 'DFL4 paired benchmark pinned runtime missing'}
if((Get-Process -Id $PID).SessionId -eq 0) {throw 'DFL4 paired benchmark requires interactive GPU desktop'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count) {throw 'Concurrent Godot process'}
Add-Type -AssemblyName System.Windows.Forms
$screen=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds
if($screen.Width -lt 1920 -or $screen.Height -lt 1080) {throw 'DFL4 paired 1080p desktop missing'}
if(![IO.Path]::IsPathRooted($OutputRoot)) {$OutputRoot=Join-Path $root $OutputRoot}
$report=Join-Path $OutputRoot ('pair-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
$cache=Join-Path $project '.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    "res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$completed=@()
foreach($case in @('off','on')){
    $dir=Join-Path $report $case
    $worlds=Join-Path $dir 'worlds'
    New-Item -ItemType Directory -Force $worlds | Out-Null
    $env:V3_WORLD_ROOT=$worlds
    $env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
    $env:V3_WORLD_ID="dfl4_pair_$case"
    $env:V3_WORLD_SEED='20261119'
    $env:V3_GEOLOGY_PROFILE='earth:temperate'
    $env:V3_CAVE_PROFILE='karst:natural'
    $env:V3_CAVE_SPAWN='90,22,20'
    if($case -eq 'on') {$env:DFL4_DOMAIN_MODE='1'} else {$env:DFL4_DOMAIN_MODE='0'}
    # Flow stays enabled for both runs. Only the DFL4 *domain classifier*
    # toggles; geometry, seed, brush positions and timing remain identical.
    $env:DFL3_MODE='survey_on'
    $env:DFL4_NORMAL_BRUSH=$(if($BrushMode -eq 'normal'){'1'}else{'0'})
    $expectedEdits=$(if($BrushMode -eq 'normal'){13}else{4})
    $env:DFL3_JSON=Join-Path $dir 'metadata.json'
    $env:DFL3_CSV=Join-Path $dir 'frames.csv'
    $env:DFL3_SCREENSHOT_ROOT=$dir
    $stdout=Join-Path $dir 'stdout.txt'
    $stderr=Join-Path $dir 'stderr.txt'
    Write-Host "DFL4_PAIR_START case=$case mode=$env:DFL4_DOMAIN_MODE"
    $p=Start-Process -FilePath $godot -ArgumentList @(
       '--path',('"'+$project+'"'),'--rendering-method','gl_compatibility',
       '--script','res://tests/dfl3_game_harness.gd'
    ) -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $null=$p.Handle
    if(!$p.WaitForExit(120000)){
       $p.Kill();$p.WaitForExit()
       throw "DFL4_PAIR_TIMEOUT case=$case report=$dir"
    }
    $p.WaitForExit()
    Write-Host "DFL4_PAIR_EXIT case=$case code=$($p.ExitCode)"
    Get-Content -LiteralPath $stdout | Select-Object -Last 8
    Get-Content -LiteralPath $stderr | Select-Object -Last 8
    if($null -eq $p.ExitCode -or $p.ExitCode -ne 0 -or
       !(Test-Path -LiteralPath $env:DFL3_CSV) -or
       !(Test-Path -LiteralPath $env:DFL3_JSON) -or
       !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL3_GAME_FIXTURE_PASS') -or
       (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:')){
       throw "DFL4_PAIR_GAMEPLAY_FAIL case=$case report=$dir"
    }
    $meta=Get-Content -LiteralPath $env:DFL3_JSON -Raw|ConvertFrom-Json
    if($meta.status -ne 'PASS' -or $meta.frames -lt 1000 -or
       $meta.edits_accepted -ne $expectedEdits -or
       $meta.edits_actually_accepted -le 0 -or
       ($meta.edits_actually_accepted+$meta.edits_legitimate_no_effect) -ne $expectedEdits -or
       !$meta.native_snapshot.ledger_exact) {
       throw "DFL4_PAIR_EVIDENCE_FAIL case=$case report=$dir"
    }
    $completed+=$case
}
$environment=[ordered]@{
  commit=(& git -C $root rev-parse HEAD).Trim()
  native_sha256=(Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
  godot_sha256=(Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash
  cpu=@(Get-CimInstance Win32_Processor | ForEach-Object Name)
  gpu=@(Get-CimInstance Win32_VideoController | ForEach-Object {"$($_.Name)/$($_.DriverVersion)"})
  resolution='1920x1080'
  renderer='GL Compatibility'
  warmup_s=12
  measured_s=34
  seed=20261119
  scenarios=@($completed)
  comparison='same finite-fluid workload, DFL4_DOMAIN_MODE only difference'
  workload=$(if($BrushMode -eq 'normal'){'13 matched normal 1.5m player remove-only VoxelTool edits forming actual finite recipient'}else{'four historical matched 6m remove-only SDF edits'})
  brush_radius_m=$(if($BrushMode -eq 'normal'){1.5}else{6.0})
  limitations=@('frame-start intervals, not true DXGI present timestamps','domain classifier ON/OFF only: identical active DFL3 flow on both sides; no mouse hardware raycast')
}
$environment|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $report 'environment.json') -Encoding UTF8
& python.exe (Join-Path $root 'scripts/dfl4_reduce.py') --root $report
if($LASTEXITCODE -ne 0){throw "DFL4_PAIR_BENCHMARK_FAIL report=$report"}
Write-Host "DFL4_PAIR_BENCHMARK_PASS report=$report"
