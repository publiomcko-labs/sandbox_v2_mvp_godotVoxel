param([ValidateSet('flat','basin')][string]$Scenario='basin')
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $engine) -or !(Test-Path $dll)){throw 'Missing engine or native'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'Interactive GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Concurrent Godot'}
$dir=Join-Path $root ('reports/generated/dfl4r-t5/'+$Scenario+'-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $dir 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $dir 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='dfl4r_t5_'+$Scenario
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:DFL4_DOMAIN_MODE='1'
$env:DFL4_DIAGNOSTIC_ROOT=$dir
$env:DFL4R_T5_SCENARIO=$Scenario
$env:DFL4R_JSON=Join-Path $dir 'metadata.json'
$env:DFL4R_OUTPUT=$dir
$stdout=Join-Path $dir 'stdout.txt'
$stderr=Join-Path $dir 'stderr.txt'
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','--script','res://tests/dfl4r_t5_gpu_harness.gd') -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$null=$p.Handle
$done=$false
$deadline=(Get-Date).AddMinutes(6)
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(2000)){$done=$true;break}
    if((Test-Path $stderr) -and (Select-String -LiteralPath $stderr -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){
        $p.Kill();$p.WaitForExit();throw "DFL4R_T5_SCRIPT_ERROR dir=$dir"
    }
}
if(!$done){$p.Kill();$p.WaitForExit();throw "DFL4R_T5_TIMEOUT dir=$dir"}
$p.WaitForExit()
Get-Content $stdout|Select-Object -Last 10
Get-Content $stderr|Select-Object -Last 10
if(!(Test-Path $env:DFL4R_JSON)){throw "T5_METADATA_MISSING dir=$dir"}
$meta=Get-Content -LiteralPath $env:DFL4R_JSON -Raw|ConvertFrom-Json
if($p.ExitCode -ne 0 -or $meta.status -ne 'PASS' -or !$meta.last_snapshot.ledger_exact -or $meta.t5_suspended -ne 0 -or $meta.t5_sdf_checks -le 0 -or !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL4R_T5_GPU_PASS')){
    throw ("DFL4R_T5_FAILED scenario="+$Scenario+" reason="+$meta.reason+" dir="+$dir)
}
if($Scenario -eq 'basin' -and ($meta.t5_pool -lt 1000 -or $meta.t5_drops -le 0)){throw "T5_BASIN_GATE_FAILED dir=$dir"}
if($Scenario -eq 'flat' -and $meta.t5_flat -le 0){throw "T5_FLAT_GATE_FAILED dir=$dir"}
Write-Host ("DFL4R_T5_GPU_SCOPED_PASS scenario="+$Scenario+" dir="+$dir)
