param([string]$OutputRoot='reports/generated/dfl4r-r5-t3')
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if((Get-Process -Id $PID).SessionId -eq 0){throw 'Interactive Windows GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Concurrent Godot process'}
$godot=Join-Path $root '.tools/godot.exe'
if(!(Test-Path $godot) -or !(Test-Path (Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'))){throw 'Native runtime missing'}
if(![IO.Path]::IsPathRooted($OutputRoot)){$OutputRoot=Join-Path $root $OutputRoot}
$dir=Join-Path $OutputRoot ('attempt-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $dir 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    "res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $dir 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='dfl4r_gpu_r5'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:DFL4_DOMAIN_MODE='1'
$env:DFL4R_R5_ROOT=$dir
$env:DFL4R_R5_JSON=Join-Path $dir 'metadata.json'
$stdout=Join-Path $dir 'stdout.txt'
$stderr=Join-Path $dir 'stderr.txt'
$p=Start-Process -FilePath $godot -ArgumentList @('--path',
    ('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility',
    '--script','res://tests/r5_t3_diagnostic_harness.gd') -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$null=$p.Handle
$deadline=(Get-Date).AddMinutes(6)
$done=$false
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(2000)){$done=$true;break}
    if((Test-Path $stderr) -and (Select-String -LiteralPath $stderr -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:' -Quiet)){
        $p.Kill();$p.WaitForExit();throw "R5_SCRIPT_ERROR dir=$dir"
    }
}
if(!$done){$p.Kill();$p.WaitForExit();throw "R5_TIMEOUT dir=$dir"}
$p.WaitForExit()
Get-Content $stdout|Select-Object -Last 12
Get-Content $stderr|Select-Object -Last 12
if($p.ExitCode -ne 0 -or !(Test-Path $env:DFL4R_R5_JSON) -or
    !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL4R_GPU_R5_T3_DIAGNOSTIC_ONLY')){
    throw "R5_GPU_E2E_FAIL dir=$dir"
}
$meta=Get-Content -LiteralPath $env:DFL4R_R5_JSON -Raw|ConvertFrom-Json
if($meta.status -ne 'DIAGNOSTIC_ONLY' -or $meta.full_R5_gate -ne 'NOT_EXECUTED' -or !($meta.diagnostic.PSObject.Properties.Name -contains 'recertification_synced') -or !$meta.ledger_exact){throw "T3_GPU_EVIDENCE_INCOMPLETE dir=$dir"}
Write-Host "DFL4R_GPU_R5_T3_DIAGNOSTIC_CAPTURED dir=$dir"
