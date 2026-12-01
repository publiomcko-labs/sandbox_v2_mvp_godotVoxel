param([string]$OutputRoot='reports/generated/dfl4r-t4b')
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$repo=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if((Get-Process -Id $PID).SessionId -eq 0){throw 'Interactive Windows GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Godot process already running'}
$godot=Join-Path $repo '.tools/godot.exe'
if(!(Test-Path $godot) -or !(Test-Path (Join-Path $repo 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'))){throw 'Pinned runtime missing'}
if(![IO.Path]::IsPathRooted($OutputRoot)){$OutputRoot=Join-Path $repo $OutputRoot}
$dir=Join-Path $OutputRoot ('attempt-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $dir 'worlds')|Out-Null
$cache=Join-Path $repo 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
  "res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $dir 'worlds'
$env:V3_MOD_ROOT=Join-Path $repo 'examples/v3/mods'
$env:V3_WORLD_ID='dfl4r_gpu_t4b'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:DFL4_DOMAIN_MODE='1'
$env:DFL4R_R5_TRACE='1'
$env:DFL4R_T4B_JSON=Join-Path $dir 'metadata.json'
$stdout=Join-Path $dir 'stdout.txt'
$stderr=Join-Path $dir 'stderr.txt'
$p=Start-Process -FilePath $godot -ArgumentList @('--path',
    ('"'+(Join-Path $repo 'godot')+'"'),'--rendering-method','gl_compatibility',
    '--script','res://tests/r5_t4b_partial_gpu_harness.gd') -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$null=$p.Handle
$deadline=(Get-Date).AddMinutes(6)
$done=$false
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(2000)){$done=$true;break}
    if((Test-Path $stderr) -and (Select-String -LiteralPath $stderr -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:' -Quiet)){
        $p.Kill();$p.WaitForExit();throw "T4B_SCRIPT_ERROR dir=$dir"
    }
}
if(!$done){$p.Kill();$p.WaitForExit();throw "T4B_TIMEOUT dir=$dir"}
$p.WaitForExit()
Get-Content $stdout|Select-Object -Last 18
Get-Content $stderr|Select-Object -Last 18
if(!(Test-Path $env:DFL4R_T4B_JSON)){throw "T4B_METADATA_MISSING dir=$dir"}
$meta=Get-Content -LiteralPath $env:DFL4R_T4B_JSON -Raw|ConvertFrom-Json
if($p.ExitCode -ne 0 -or $meta.status -ne 'POSITIVE_PARTIAL_SDF_FIFO_REFUGE_AND_FLOW_PASS' -or
   $meta.evidence.moved_litres -le 0 -or !$meta.evidence.owner_mass_delta_matches_link -or
   !$meta.evidence.post_sdf_corridor_open -or !$meta.evidence.still_open -or
   !$meta.evidence.resumed_advection -or !$meta.ledger_exact -or
   !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL4R_GPU_T4B_POSITIVE_PARTIAL_FIFO_SDF_PASS')){
    throw "T4B_GPU_E2E_FAIL dir=$dir"
}
Write-Host "DFL4R_GPU_T4B_PASS dir=$dir"
