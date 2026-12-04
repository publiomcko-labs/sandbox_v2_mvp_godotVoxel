param([ValidateSet('baseline','candidate')][string]$Mode,[ValidateSet(1,10)][int]$Scale)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $engine) -or !(Test-Path $dll)){throw 'RPL2 runtime missing'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'RPL2 real interactive GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Concurrent Godot process'}
$reportRoot='reports/generated/g21-relay-rev7-closure/'+$Mode+'-'+$Scale+'x/'
$run=Join-Path $root ($reportRoot+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $run 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $run 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='g21_rev7_closure_'+$Mode
$env:G20_HALO_DISABLED='0'
$env:G21_COMPARE_MODE=$Mode
$env:RPL3_STRESS_SCALE="$Scale"
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:RPL2_DIAGNOSTIC_ROOT=$run
$env:RPL2_GPU_JSON=Join-Path $run 'metadata.json'
$env:G21_REV7_CLOSURE_FIXTURE=Join-Path $root 'docs/fixtures/rpl3_human_20261203_rev7_edits.json'
if((Get-FileHash $env:G21_REV7_CLOSURE_FIXTURE -Algorithm SHA256).Hash -ne 'BE9A2A1ADBC77C2D821824F05B250A5E5A8FC9CF9AF4F835C3150F38B87F45F6'){throw 'Complementary fixture hash mismatch'}
$env:RPL2_RUNTIME_SHA=$env:G20_RUNTIME_SHA
$env:RPL2_NATIVE_SHA256=(Get-FileHash $dll -Algorithm SHA256).Hash
$env:RPL2_GODOT_SHA256=(Get-FileHash $engine -Algorithm SHA256).Hash
$out=Join-Path $run 'stdout.txt'
$err=Join-Path $run 'stderr.txt'
$testScript='res://tests/rpl3_g21_relay_rev7_closure.gd'
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','--script',$testScript) -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$deadline=(Get-Date).AddMinutes(16)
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
if($p.ExitCode -ne 0 -or $m.status -ne 'PASS' -or !$m.final.ledger_exact -or !$m.F9 -or !(Select-String -LiteralPath $out -SimpleMatch 'G21_RELAY_FOCAL_OBSERVATION')){throw "G21_FOCAL_FAIL mode=$Mode reason=$($m.reason) dir=$run"}
Write-Host "G21_FOCAL_IDENTITY mode=$Mode native=$env:RPL2_NATIVE_SHA256 godot=$env:RPL2_GODOT_SHA256 dir=$run"
