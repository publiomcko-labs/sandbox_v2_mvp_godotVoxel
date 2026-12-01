param([ValidateSet(1,10)][int]$Scale=1)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $engine) -or !(Test-Path $dll)){throw 'RPL3 runtime missing'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'RPL3 real interactive GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Concurrent Godot process'}
$run=Join-Path $root ('reports/generated/rpl3-gpu/'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $run 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $run 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:RPL3_STRESS_SCALE="$Scale"
$env:V3_WORLD_ID="rpl3_gpu_$($Scale)x"
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:RPL2_DIAGNOSTIC_ROOT=$run
$env:RPL2_GPU_JSON=Join-Path $run 'metadata.json'
$pin=Get-Content -LiteralPath (Join-Path $root 'docs/V3_4_DFL_RPL3_EVALUATION_PIN.json') -Raw | ConvertFrom-Json
if($pin.status -ne 'NATIVE_PASS_GPU_PENDING' -or $pin.native_commit -notmatch '^[a-f0-9]{40}
$env:RPL2_NATIVE_SHA256=(Get-FileHash $dll -Algorithm SHA256).Hash
$env:RPL2_GODOT_SHA256=(Get-FileHash $engine -Algorithm SHA256).Hash
$out=Join-Path $run 'stdout.txt'
$err=Join-Path $run 'stderr.txt'
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','--script','res://tests/rpl3_gpu_stress.gd') -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$deadline=(Get-Date).AddMinutes(12)
$finished=$false
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(2000)){$finished=$true;break}
    if((Test-Path $err) -and (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){
        $p.Kill();$p.WaitForExit();throw "RPL3_SCRIPT_ERROR dir=$run"
    }
}
if(!$finished){$p.Kill();$p.WaitForExit();throw "RPL3_GPU_TIMEOUT dir=$run"}
$p.WaitForExit()
Get-Content $out | Select-Object -Last 20
Get-Content $err | Select-Object -Last 20
if(!(Test-Path $env:RPL2_GPU_JSON)){throw "RPL3_GPU_METADATA_MISSING dir=$run"}
$m=Get-Content -LiteralPath $env:RPL2_GPU_JSON -Raw | ConvertFrom-Json
if($p.ExitCode -ne 0 -or $m.status -ne 'PASS' -or !$m.final.ledger_exact -or !$m.emission_seen -or !$m.basin_seen -or !$m.spill_seen -or !$m.chain_seen -or !$m.F9 -or !$m.rpl3_stability -or !(Select-String -LiteralPath $out -SimpleMatch 'RPL2_REAL_GPU_PASS')){
    throw "RPL3_GPU_NOT_APPROVED reason=$($m.reason) emission=$($m.emission_seen) basin=$($m.basin_seen) spill=$($m.spill_seen) dir=$run"
}
Write-Host "RPL3_REAL_GPU_PASS scale=$Scale native=$env:RPL2_NATIVE_SHA256 godot=$env:RPL2_GODOT_SHA256 dir=$run"
){throw 'RPL3 runtime provenance not pinned'}
$env:RPL2_RUNTIME_SHA=[string]$pin.native_commit
$env:RPL2_NATIVE_SHA256=(Get-FileHash $dll -Algorithm SHA256).Hash
$env:RPL2_GODOT_SHA256=(Get-FileHash $engine -Algorithm SHA256).Hash
$out=Join-Path $run 'stdout.txt'
$err=Join-Path $run 'stderr.txt'
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','--script','res://tests/rpl3_gpu_stress.gd') -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$deadline=(Get-Date).AddMinutes(12)
$finished=$false
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(2000)){$finished=$true;break}
    if((Test-Path $err) -and (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){
        $p.Kill();$p.WaitForExit();throw "RPL3_SCRIPT_ERROR dir=$run"
    }
}
if(!$finished){$p.Kill();$p.WaitForExit();throw "RPL3_GPU_TIMEOUT dir=$run"}
$p.WaitForExit()
Get-Content $out | Select-Object -Last 20
Get-Content $err | Select-Object -Last 20
if(!(Test-Path $env:RPL2_GPU_JSON)){throw "RPL3_GPU_METADATA_MISSING dir=$run"}
$m=Get-Content -LiteralPath $env:RPL2_GPU_JSON -Raw | ConvertFrom-Json
if($p.ExitCode -ne 0 -or $m.status -ne 'PASS' -or !$m.final.ledger_exact -or !$m.emission_seen -or !$m.basin_seen -or !$m.spill_seen -or !$m.chain_seen -or !$m.F9 -or !$m.rpl3_stability -or !(Select-String -LiteralPath $out -SimpleMatch 'RPL2_REAL_GPU_PASS')){
    throw "RPL3_GPU_NOT_APPROVED reason=$($m.reason) emission=$($m.emission_seen) basin=$($m.basin_seen) spill=$($m.spill_seen) dir=$run"
}
Write-Host "RPL3_REAL_GPU_PASS scale=$Scale native=$env:RPL2_NATIVE_SHA256 godot=$env:RPL2_GODOT_SHA256 dir=$run"
