param(
    [string]$OutputRoot='reports/generated/dfl4-benchmark'
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project=Join-Path $root 'godot'
$godot=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $godot) -or !(Test-Path $dll)){throw 'DFL4R R7 pinned runtime missing'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'DFL4R R7 interactive GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'DFL4R R7 concurrent Godot process'}
Add-Type -AssemblyName System.Windows.Forms
$screen=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds
if($screen.Width -lt 1920 -or $screen.Height -lt 1080){throw 'DFL4R R7 1080p GPU required'}
if(![IO.Path]::IsPathRooted($OutputRoot)){$OutputRoot=Join-Path $root $OutputRoot}
$report=Join-Path $OutputRoot ('pair-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
$cache=Join-Path $project '.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    "res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$completed=@()
# Each case shares geometry/recipe/brushes and the exact runtime DLL.
# dfl_off: hydro solver OFF, DFL material visual mesh OFF, but SAME
# terrain-generated DFL recipe and VoxelTool SDF for strictly comparable edits.
# dfl3: solver ON, DFL4 survey OFF. dfl4: solver + DFL4 survey ON.
foreach($scenario in @('static','active')) {
  foreach($case in @('dfl_off','dfl3','dfl4')){
    $dir=Join-Path (Join-Path $report $scenario) $case
    $worlds=Join-Path $dir 'worlds'
    New-Item -ItemType Directory -Force $worlds|Out-Null
    $env:V3_WORLD_ROOT=$worlds
    $env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
    $env:V3_WORLD_ID="dfl4r_r7_$($scenario)_$($case)"
    $env:V3_WORLD_SEED='20261119'
    $env:V3_GEOLOGY_PROFILE='earth:temperate'
    $env:V3_CAVE_PROFILE='karst:natural'
    $env:V3_CAVE_SPAWN='90,22,20'
    $env:DFL4_DOMAIN_MODE=$(if($case -eq 'dfl4'){'1'}else{'0'})
    $env:DFL3_MODE=$(if($case -eq 'dfl_off'){'survey_off'}else{'survey_on'})
    $env:DFL4_BENCH_BASELINE=$(if($case -eq 'dfl_off'){'dfl_off'}else{''})
    $env:DFL4_BENCH_CASE=$(if($scenario -eq 'active'){'basin'}else{'static'})
    $env:DFL4_NORMAL_BRUSH='1'
    $expectedEdits=$(if($scenario -eq 'active'){19}else{0})
    $env:DFL3_JSON=Join-Path $dir 'metadata.json'
    $env:DFL3_CSV=Join-Path $dir 'frames.csv'
    $env:DFL3_SCREENSHOT_ROOT=$dir
    $stdout=Join-Path $dir 'stdout.txt'
    $stderr=Join-Path $dir 'stderr.txt'
    Write-Host "DFL4R_R7_START scenario=$scenario case=$case"
    $p=Start-Process -FilePath $godot -ArgumentList @(
        '--path',('"'+$project+'"'),'--rendering-method','gl_compatibility',
        '--script','res://tests/dfl3_game_harness.gd'
    ) -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $null=$p.Handle
    if(!$p.WaitForExit(120000)){
        $p.Kill();$p.WaitForExit()
        throw "DFL4R_R7_TIMEOUT scenario=$scenario case=$case dir=$dir"
    }
    $p.WaitForExit()
    Get-Content -LiteralPath $stdout|Select-Object -Last 5
    Get-Content -LiteralPath $stderr|Select-Object -Last 5
    if($p.ExitCode -ne 0 -or !(Test-Path $env:DFL3_JSON) -or
       !(Test-Path $env:DFL3_CSV) -or
       !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL3_GAME_FIXTURE_PASS') -or
       (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:')){
        throw "DFL4R_R7_GAMEPLAY_FAIL scenario=$scenario case=$case dir=$dir"
    }
    $meta=Get-Content -LiteralPath $env:DFL3_JSON -Raw|ConvertFrom-Json
    if($meta.status -ne 'PASS' -or $meta.frames -lt 1000 -or
       $meta.edits_accepted -ne $expectedEdits -or
       ($meta.edits_actually_accepted+$meta.edits_legitimate_no_effect) -ne $expectedEdits -or
       ($scenario -eq 'active' -and $meta.edits_actually_accepted -lt 1) -or
       ($case -ne 'dfl_off' -and !$meta.native_snapshot.ledger_exact) -or
       ($case -eq 'dfl_off' -and $meta.mode -ne 'survey_off')){
        throw "DFL4R_R7_EVIDENCE_FAIL scenario=$scenario case=$case dir=$dir"
    }
    $completed+=("$scenario/$case")
  }
}
$environment=[ordered]@{
  commit=(& git -C $root rev-parse HEAD).Trim()
  native_source_commit='ca874bf322a36aa599f4fbc84151e89737c99bdf'
  native_source_run=46620982873
  native_sha256=(Get-FileHash $dll -Algorithm SHA256).Hash
  godot_sha256=(Get-FileHash $godot -Algorithm SHA256).Hash
  cpu=@(Get-CimInstance Win32_Processor|ForEach-Object Name)
  gpu=@(Get-CimInstance Win32_VideoController|ForEach-Object {"$($_.Name)/$($_.DriverVersion)"})
  resolution='1920x1080'
  renderer='GL Compatibility'
  warmup_s=12
  measured_s=34
  seed=20261119
  scenarios=@($completed)
  comparison='Full DFL hydraulic+visual OFF versus DFL4 ON; separately incremental DFL3 versus DFL4'
  terrain='same DFL recipe-generated terrain, seed, geology/caves and VoxelTool SDF in all cases'
  workload='static 0 edits; active 19 identical 1.5m normal player excavations for a real finite B'
  limitations=@('frame-start intervals; not DXGI presentation timestamps',
                'DFL procedural terrain recipe retained in OFF to guarantee identical geometry')
}
$environment|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $report 'environment.json') -Encoding UTF8
& python.exe (Join-Path $root 'scripts/dfl4_reduce.py') --root $report
if($LASTEXITCODE -ne 0){throw "DFL4R_R7_FAIL report=$report"}
Write-Host "DFL4R_R7_FULL_AND_INCREMENTAL_PASS report=$report"
