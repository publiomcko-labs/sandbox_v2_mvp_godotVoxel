$Mode='candidate'; $Scale=10
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path $engine) -or !(Test-Path $dll)){throw 'RPL2 runtime missing'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'RPL2 real interactive GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){throw 'Concurrent Godot process'}
$reportRoot='reports/generated/g21-human-prolonged/'+$Mode+'-'+$Scale+'x/'
$run=Join-Path $root ($reportRoot+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $run 'worlds')|Out-Null
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $run 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='g21_human_prolonged_'+$Mode
$env:G20_HALO_DISABLED='0'
$env:G21_COMPARE_MODE=$Mode
$env:G21_HUMAN_FIXTURE=(Join-Path $root 'docs/fixtures/rpl3_human_20261204_rev37_edits.json')
$env:RPL3_STRESS_SCALE="$Scale"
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
$testScript='res://tests/rpl3_g21_r7_flow_prolonged.gd'
$p=$null
$killReason=$null
$failureReason=$null
function Save-ProcessReceipt {
    $exitCode=$null
    $processId=$null
    if($null -ne $p){
        $processId=$p.Id
        if($p.HasExited){$p.WaitForExit();$exitCode=$p.ExitCode}
    }
    [ordered]@{runtime=$env:RPL2_RUNTIME_SHA;process_id=$processId;exit_code=$exitCode;
        launcher_kill_reason=$killReason;failure_reason=$failureReason;
        metadata_present=(Test-Path -LiteralPath $env:RPL2_GPU_JSON);
        stdout_present=(Test-Path -LiteralPath $out);stderr_present=(Test-Path -LiteralPath $err);
        utc=[DateTimeOffset]::UtcNow.ToString('o')} |
        ConvertTo-Json | Set-Content -LiteralPath (Join-Path $run 'process_exit.json') -Encoding UTF8
    Write-Host "RPL2_PROCESS_EXIT_CODE=$exitCode metadata_present=$(Test-Path -LiteralPath $env:RPL2_GPU_JSON) launcher_kill=$killReason"
}
try {
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"'+(Join-Path $root 'godot')+'"'),'--rendering-method','gl_compatibility','--script',$testScript) -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$deadline=(Get-Date).AddMinutes(150)
$finished=$false
while((Get-Date) -lt $deadline){
    if($p.WaitForExit(2000)){$finished=$true;break}
    if((Test-Path $err) -and (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){
        $killReason="SCRIPT_ERROR";$p.Kill();$p.WaitForExit();throw "RPL2_SCRIPT_ERROR dir=$run"
    }
}
if(!$finished){$killReason="TIMEOUT";$p.Kill();$p.WaitForExit();throw "RPL2_GPU_TIMEOUT dir=$run"}
$p.WaitForExit()
# Independent process receipt is written before any metadata-dependent gate.
Save-ProcessReceipt
Get-Content $out | Select-Object -Last 20
Get-Content $err | Select-Object -Last 20
if(!(Test-Path $env:RPL2_GPU_JSON)){throw "RPL2_GPU_METADATA_MISSING dir=$run"}
$m=Get-Content -LiteralPath $env:RPL2_GPU_JSON -Raw | ConvertFrom-Json
if($p.ExitCode -ne 0 -or !$m.diagnostic_only -or !$m.final.ledger_exact -or !$m.F9){throw "G21_DIAGNOSTIC_INTERRUPTED reason=$($m.reason) dir=$run"}
if($m.diagnostic_outcome -notin @('DIAGNOSTIC_SILL_CERTIFIED','DIAGNOSTIC_NO_SILL_600S','DIAGNOSTIC_TARGET_UNRESOLVED')){throw "Unexpected diagnostic outcome: $($m.diagnostic_outcome)"}
Write-Host "G21_PROLONGED_OUTCOME=$($m.diagnostic_outcome) sim=$($m.diagnostic_last_sim_s) native=$env:RPL2_NATIVE_SHA256 godot=$env:RPL2_GODOT_SHA256"
}
catch {
    $failureReason=$_.Exception.Message
    $exitCode=$null
    if($null -ne $p -and $p.HasExited){$p.WaitForExit();$exitCode=$p.ExitCode}
    @{reason=$failureReason;runtime=$env:RPL2_RUNTIME_SHA;exit_code=$exitCode;
        launcher_kill_reason=$killReason;metadata_present=(Test-Path -LiteralPath $env:RPL2_GPU_JSON);
        utc=[DateTimeOffset]::UtcNow.ToString('o')} |
        ConvertTo-Json | Set-Content (Join-Path $run 'interruption.json') -Encoding UTF8
    throw
}
finally {
    if($null -ne $p -and !$p.HasExited){
        if(!$killReason){$killReason="FINALLY_CLEANUP"}
        $p.Kill();$p.WaitForExit()
    }
    Save-ProcessReceipt
}
