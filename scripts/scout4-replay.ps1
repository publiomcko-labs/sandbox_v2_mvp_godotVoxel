param([string]$Edits='docs/fixtures/scout_edits_20261225_session1.jsonl',[int]$SimEnd=200)
# PROPOSED / NOT_AUTHORIZED. Replays recorded player edits on the graph-owned water mode; prints the telemetry.
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $engine) -or !(Test-Path $dll)){throw 'Runtime missing'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){Write-Warning 'Concurrent Godot process present (allowed)'}
$run=Join-Path $root ('reports/generated/scout4-replay/'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $run 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $run 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='scout4_replay'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:G20_HALO_DISABLED='0'
$env:RPL3_STRESS_SCALE='1'
$env:RPL2_DIAGNOSTIC_ROOT=$run
$env:SCOUT_SUBSTITUTE='1'
$env:SCOUT_LIVE_LOG=Join-Path $run 'scout_live.jsonl'
$env:SCOUT_REPLAY_EDITS=(Resolve-Path (Join-Path $root $Edits)).Path
$env:SCOUT_REPLAY_SIM_END="$SimEnd"
$out=Join-Path $run 'stdout.txt'
$err=Join-Path $run 'stderr.txt'
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','--script','res://tests/scout_edit_replay.gd') -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
if(!$p.WaitForExit(20*60000)){$p.Kill();$p.WaitForExit();Write-Host 'SCOUT4_REPLAY_TIMEOUT'}
Write-Host "SCOUT4_REPLAY_EXIT code=$($p.ExitCode)"
if(Test-Path $env:SCOUT_LIVE_LOG){Get-Content $env:SCOUT_LIVE_LOG | ForEach-Object { Write-Host ('SCOUT_LIVE '+$_) }}
Get-Content $out -ErrorAction SilentlyContinue | Select-String 'SCOUT_REPLAY' | ForEach-Object { Write-Host $_.Line }
Get-Content $err -ErrorAction SilentlyContinue | Select-Object -Last 15 | ForEach-Object { Write-Host "ERR $_" }
