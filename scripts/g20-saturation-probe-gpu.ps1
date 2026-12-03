param([switch]$TemporalFocal)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $engine) -or !(Test-Path $dll)){throw 'RPL2 runtime missing'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'RPL2 real interactive GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Concurrent Godot process'}
$reportRoot=if($TemporalFocal){'reports/generated/rpl3-g20-gpu/'}else{'reports/generated/rpl2-gpu/'}
$run=Join-Path $root ($reportRoot+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $run 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $run 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='rpl2_gpu'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:RPL2_DIAGNOSTIC_ROOT=$run
$env:RPL2_GPU_JSON=Join-Path $run 'metadata.json'
$env:RPL2_RUNTIME_SHA=$env:G20_RUNTIME_SHA
$env:RPL2_NATIVE_SHA256=(Get-FileHash $dll -Algorithm SHA256).Hash
$env:RPL2_GODOT_SHA256=(Get-FileHash $engine -Algorithm SHA256).Hash
$out=Join-Path $run 'stdout.txt'
$err=Join-Path $run 'stderr.txt'
$testScript=if($TemporalFocal){'res://tests/rpl3_g20_temporal_gpu.gd'}else{'res://tests/rpl3_g20_saturation_probe_gpu.gd'}
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','--script',$testScript) -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$deadline=(Get-Date).AddMinutes(12)
$finished=$false
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(2000)){$finished=$true;break}
    if((Test-Path $err) -and (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){
        $p.Kill();$p.WaitForExit();throw "RPL2_SCRIPT_ERROR dir=$run"
    }
}
if(!$finished){$p.Kill();$p.WaitForExit();throw "RPL2_GPU_TIMEOUT dir=$run"}
$p.WaitForExit()
Get-Content $out | Select-Object -Last 20
Get-Content $err | Select-Object -Last 20
if(!(Test-Path $env:RPL2_GPU_JSON)){throw "RPL2_GPU_METADATA_MISSING dir=$run"}
$m=Get-Content -LiteralPath $env:RPL2_GPU_JSON -Raw | ConvertFrom-Json
if($TemporalFocal){
    if($p.ExitCode -ne 0 -or $m.status -ne 'PASS' -or !$m.final.ledger_exact -or !$m.emission_seen -or !$m.g20_floor_verified -or !$m.F9 -or $m.g20_selected -le 0 -or !(Select-String -LiteralPath $out -SimpleMatch 'G20_1_REAL_GPU_PASS')){
        throw "G20_1_GPU_NOT_APPROVED reason=$($m.reason) dir=$run"
    }
    Write-Host "G20_1_GPU_PASS native=$env:RPL2_NATIVE_SHA256 godot=$env:RPL2_GODOT_SHA256 dir=$run"
    exit 0
}
if($p.ExitCode -ne 0 -or $m.status -ne 'PASS' -or !$m.final.ledger_exact -or !$m.emission_seen -or !$m.basin_seen -or !$m.spill_seen -or !$m.F9 -or !(Select-String -LiteralPath $out -SimpleMatch 'RPL2_REAL_GPU_PASS')){
    throw "RPL2_GPU_NOT_APPROVED reason=$($m.reason) emission=$($m.emission_seen) basin=$($m.basin_seen) spill=$($m.spill_seen) dir=$run"
}
Write-Host "RPL2_REAL_GPU_PASS native=$env:RPL2_NATIVE_SHA256 godot=$env:RPL2_GODOT_SHA256 dir=$run"
