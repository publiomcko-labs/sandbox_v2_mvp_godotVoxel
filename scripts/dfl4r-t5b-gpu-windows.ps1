param()
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$godot=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $godot) -or !(Test-Path $dll)){throw 'Pinned runtime missing'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'Interactive GPU desktop required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Concurrent Godot process'}
$dir=Join-Path $root ('reports/generated/dfl4r-t5b/'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $dir 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $dir 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='dfl4r_t5b_long_unknown_cave'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:DFL4_DOMAIN_MODE='1'
$env:DFL4_DIAGNOSTIC_ROOT=$dir
$env:DFL4R_T5B_JSON=Join-Path $dir 'metadata.json'
$out=Join-Path $dir 'stdout.txt'
$err=Join-Path $dir 'stderr.txt'
$p=Start-Process -FilePath $godot -ArgumentList @('--path',('\"'+(Join-Path $root 'godot')+'\"'),'--rendering-method','gl_compatibility','--script','res://tests/dfl4r_t5b_gpu_harness.gd') -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$done=$false
$deadline=(Get-Date).AddMinutes(10)
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(2000)){$done=$true;break}
    if((Test-Path $err) -and (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){
        $p.Kill();$p.WaitForExit();throw "T5B_SCRIPT_ERROR dir=$dir"
    }
}
if(!$done){$p.Kill();$p.WaitForExit();throw "T5B_PROCESS_TIMEOUT dir=$dir"}
$p.WaitForExit()
Get-Content $out|Select-Object -Last 16
Get-Content $err|Select-Object -Last 12
if(!(Test-Path $env:DFL4R_T5B_JSON)){throw "T5B_METADATA_MISSING dir=$dir"}
$m=Get-Content -LiteralPath $env:DFL4R_T5B_JSON -Raw|ConvertFrom-Json
if($p.ExitCode -ne 0 -or $m.status -ne 'PASS' -or !$m.final.ledger_exact -or $m.max_wet_reach_m -le 47 -or !$m.resume_without_edit -or !$m.cave_isolated -or !$m.unknown_seen -or !(Select-String -LiteralPath $out -SimpleMatch 'DFL4R_T5B_GPU_PASS')){
    throw ("T5B_GPU_FAILED reason="+$m.reason+" wet_m="+$m.max_wet_reach_m+" unknown="+$m.unknown_seen+" resume="+$m.resume_without_edit+" dir="+$dir)
}
Write-Host ("DFL4R_T5B_GPU_PASS dir="+$dir)
