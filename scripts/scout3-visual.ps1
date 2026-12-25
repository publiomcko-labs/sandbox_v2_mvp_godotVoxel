param([int]$MaxMinutes=60,[switch]$NoSubstitute)
# PROPOSED / NOT_AUTHORIZED. Interactive visual session of the scout/link graph-owned water mode.
# Human acceptance: NOT_ISSUED. Requires a built runtime (scripts/bootstrap-windows.ps1) on an interactive desktop.
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $engine) -or !(Test-Path $dll)){throw 'Runtime missing: run scripts/bootstrap-windows.ps1 first'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'Interactive desktop required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){Write-Warning 'Concurrent Godot process present (allowed)'}
$run=Join-Path $root ('reports/generated/scout3-visual/'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $run 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $run 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='scout3_visual'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:G20_HALO_DISABLED='0'
$env:RPL3_STRESS_SCALE='1'
$env:RPL2_DIAGNOSTIC_ROOT=$run
if(!$NoSubstitute){$env:SCOUT_SUBSTITUTE='1'}
$env:SCOUT_LIVE_LOG=Join-Path $run 'scout_live.jsonl'
$env:SCOUT_EDIT_LOG=Join-Path $run 'scout_edits.jsonl'
$out=Join-Path $run 'stdout.txt'
$err=Join-Path $run 'stderr.txt'
Write-Host "SCOUT3_VISUAL_START substitute=$env:SCOUT_SUBSTITUTE dir=$run (close the game window to finish; auto-close after $MaxMinutes min)"
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','res://scenes/v3_rpl2_main.tscn') -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
if(!$p.WaitForExit($MaxMinutes*60000)){$p.Kill();$p.WaitForExit();Write-Host 'SCOUT3_VISUAL_AUTOCLOSE'}
Write-Host "SCOUT3_VISUAL_EXIT code=$($p.ExitCode)"
if(Test-Path $env:SCOUT_LIVE_LOG){Get-Content $env:SCOUT_LIVE_LOG | Select-Object -Last 400 | ForEach-Object { Write-Host ('SCOUT_LIVE '+$_) }}
if(Test-Path $env:SCOUT_EDIT_LOG){Get-Content $env:SCOUT_EDIT_LOG | ForEach-Object { Write-Host ('SCOUT_EDIT '+$_) }}
Get-Content $out -ErrorAction SilentlyContinue | Select-String 'SCOUT|RPL2_GAME' | Select-Object -Last 20 | ForEach-Object { Write-Host $_.Line }
Get-Content $err -ErrorAction SilentlyContinue | Select-Object -Last 15 | ForEach-Object { Write-Host "ERR $_" }
