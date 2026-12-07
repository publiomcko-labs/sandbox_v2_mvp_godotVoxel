param()
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$run=$PSScriptRoot
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$fixture=Join-Path $root 'docs/fixtures/rpl3_human_20261204_rev37_edits.json'
if((Get-Process -Id $PID).SessionId -eq 0){throw 'interactive desktop GPU required by the original Human37 harness'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Concurrent local Godot process'}
$active=@(& gh run list --repo publiomcko-labs/sandbox_v2_mvp_godotVoxel --branch exp/v3-reservoir-parcels --status in_progress --json databaseId,name,status,headSha | ConvertFrom-Json)
if($active.Count){throw "Runner GPU/Actions job active: $($active | ConvertTo-Json -Compress)"}
if(!(Test-Path $engine) -or !(Test-Path $fixture) -or !(Test-Path $dll)){throw 'Missing Godot engine, fixture or Native DLL'}
$env:V3_WORLD_ROOT=Join-Path $run 'worlds'
New-Item -ItemType Directory -Force $env:V3_WORLD_ROOT | Out-Null
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='g21_wet51_52_human37_diag'
$env:G20_HALO_DISABLED='0'
$env:G21_COMPARE_MODE='candidate'
$env:G21_HUMAN_FIXTURE=$fixture
$env:RPL3_STRESS_SCALE='10'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:RPL2_DIAGNOSTIC_ROOT=$run
$env:RPL2_GPU_JSON=Join-Path $run 'metadata.json'
$env:G20_RUNTIME_SHA='2c41c8c2d559d97b8d59ccdd126d97dd389c1d49'
$env:RPL2_RUNTIME_SHA=$env:G20_RUNTIME_SHA
$env:RPL2_NATIVE_SHA256=(Get-FileHash $dll -Algorithm SHA256).Hash
$env:RPL2_GODOT_SHA256=(Get-FileHash $engine -Algorithm SHA256).Hash
$env:RPL2_OWNER99_FLOW_CAPTURE=Join-Path $run 'wet51-52-diagnostic.raw.jsonl'
$out=Join-Path $run 'stdout.txt'
$err=Join-Path $run 'stderr.txt'
$testScript='res://tests/rpl3_g21_human_rev37_wet_diag.gd'
$commandLine="--path `"$(Join-Path $root 'godot')`" --rendering-method gl_compatibility --script $testScript"
[IO.File]::WriteAllText((Join-Path $run 'command.txt'),$commandLine+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','--script',$testScript) -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$deadline=(Get-Date).AddMinutes(60)
$finished=$false
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(30000)){$finished=$true;break}
    $raw_bytes=if(Test-Path $env:RPL2_OWNER99_FLOW_CAPTURE){(Get-Item -LiteralPath $env:RPL2_OWNER99_FLOW_CAPTURE).Length}else{0}
    Write-Host "Human37 active; JSONL bytes=$raw_bytes; process=$($p.Id); $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
    if((Test-Path $err) -and (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){
        $p.Kill();$p.WaitForExit();throw "RPL2_SCRIPT_ERROR dir=$run"
    }
}
if(!$finished){$p.Kill();$p.WaitForExit();throw "RPL2_GPU_TIMEOUT dir=$run"}
$p.WaitForExit()
$reason='metadata missing'
if(Test-Path $env:RPL2_GPU_JSON){$m=Get-Content -LiteralPath $env:RPL2_GPU_JSON -Raw | ConvertFrom-Json;$reason=[string]$m.reason}
$summary=[ordered]@{
    runtime_reference=$env:G20_RUNTIME_SHA
    diagnostic_native_sha256=$env:RPL2_NATIVE_SHA256
    godot_sha256=$env:RPL2_GODOT_SHA256
    fixture=$fixture
    fixture_sha256=(Get-FileHash $fixture -Algorithm SHA256).Hash
    seed=20261119;edits=37;revision_expected=37;scale=10;horizon_sim_s=282.75
    command=$commandLine;exit_code=$p.ExitCode;reason=$reason
    capture_bytes=if(Test-Path $env:RPL2_OWNER99_FLOW_CAPTURE){(Get-Item -LiteralPath $env:RPL2_OWNER99_FLOW_CAPTURE).Length}else{0}
    run=$run
}
[IO.File]::WriteAllText((Join-Path $run 'execution-summary.json'),($summary|ConvertTo-Json -Depth 8), (New-Object Text.UTF8Encoding($false)))
Get-Content $out | Select-Object -Last 16
Get-Content $err | Select-Object -Last 16
$summary | ConvertTo-Json -Depth 8
if(!(Test-Path $env:RPL2_GPU_JSON)){throw "RPL2_GPU_METADATA_MISSING dir=$run"}
if($reason -ne 'OWNER_RECOVERY_ORIGINAL_HORIZON'){throw "OWNER99_FLOW_CAPTURE_UNEXPECTED_REASON=$reason dir=$run"}
