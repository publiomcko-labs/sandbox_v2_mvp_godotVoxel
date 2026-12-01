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
if(!(Test-Path $godot) -or !(Test-Path $dll)){throw 'DFL4R R7 missing pinned runtime'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'DFL4R R7 interactive GPU required'}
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
foreach($scenario in @('static','active')) {
  foreach($case in @('off','on')){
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
    $env:DFL4_DOMAIN_MODE=$(if($case -eq 'on'){'1'}else{'0'})
    $env:DFL3_MODE='survey_on'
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
    Get-Content -LiteralPath $stdout|Select-Object -Last 7
    Get-Content -LiteralPath $stderr|Select-Object -Last 7
    if($p.ExitCode -ne 0 -or !(Test-Path $env:DFL3_JSON) -or
       !(Test-Path $env:DFL3_CSV) -or
       !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL3_GAME_FIXTURE_PASS') -or
       (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:')){
        throw "DFL4R_R7_GAMEPLAY_FAIL scenario=$scenario case=$case dir=$dir"
    }
    $meta=Get-Content -LiteralPath $env:DFL3_JSON -Raw|ConvertFrom-Json
    if($meta.status -ne 'PASS' -or $meta.frames -lt 1000 -or
       $meta.edits_accepted -ne $expectedEdits -or
       $meta.edits_actually_accepted+$meta.edits_legitimate_no_effect -ne $expectedEdits -or
       ($scenario -eq 'active' -and $meta.edits_actually_accepted -lt 1) -or
       !$meta.native_snapshot.ledger_exact){
        throw "DFL4R_R7_EVIDENCE_FAIL scenario=$scenario case=$case dir=$dir"
    }
    $completed+=("$scenario/$case")
  }
}
$environment=[ordered]@{
  commit=(& git -C $root rev-parse HEAD).Trim()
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
  comparison='static+active matched pairs; DFL4 classifier ON/OFF with DFL3 base active'
  workload='static no edits; active 19 identical SDF-known 1.5m player excavations for real finite B'
  limits='R7 incremental DFL4-versus-DFL3 only; full DFL-off baseline remains separately required'
}
$environment|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $report 'environment.json') -Encoding UTF8
& python.exe (Join-Path $root 'scripts/dfl4_reduce.py') --root $report
if($LASTEXITCODE -ne 0){throw "DFL4R_R7_FAIL report=$report"}
Write-Host "DFL4R_R7_INCREMENTAL_PASS report=$report"
