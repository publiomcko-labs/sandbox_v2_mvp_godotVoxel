param([Parameter(Mandatory=$true)][string]$Mode,[Parameter(Mandatory=$true)][string]$Project,[Parameter(Mandatory=$true)][string]$WorldRoot,[Parameter(Mandatory=$true)][string]$OutDir,[Parameter(Mandatory=$true)][string]$Engine,[Parameter(Mandatory=$true)][string]$ModRoot)
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force -Path $WorldRoot,$OutDir | Out-Null
$report=Join-Path $OutDir "$Mode-report.json"
$stdout=Join-Path $OutDir "$Mode-stdout.log"
$stderr=Join-Path $OutDir "$Mode-stderr.log"
$monitor=Join-Path $OutDir "$Mode-process-monitor.jsonl"
$env:V3_MOD_ROOT=$ModRoot
$env:V3_WORLD_ROOT=$WorldRoot
$env:V3_WORLD_ID='rf22de_95_edit_paired'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:RF22B_MODE=$Mode
$env:RF22B_NATIVE_REPORT=$report
Remove-Item Env:RF22B_NATIVE_TRACE_PATH -ErrorAction SilentlyContinue
foreach($name in @('R9_G2A','R9_G2B','R9_G2C','R9_G2D','R9_G2E','R9_G2F')){Remove-Item "Env:$name" -ErrorAction SilentlyContinue}
$arguments=@('--path',$Project,'--rendering-method','gl_compatibility','--script','res://tests/rf22de_integrated_95.gd')
$p=Start-Process -FilePath $Engine -ArgumentList $arguments -WorkingDirectory $Project -PassThru -WindowStyle Hidden -RedirectStandardOutput $stdout -RedirectStandardError $stderr
while(-not $p.HasExited){
    $p.Refresh()
    if(-not $p.HasExited){
        $load=$null
        try{$load=[math]::Round((Get-CimInstance Win32_Processor | Measure-Object LoadPercentage -Average).Average,1)}catch{}
        $workers=(Get-Process Runner.Worker -ErrorAction SilentlyContinue | Measure-Object).Count
        $row=[ordered]@{utc=[DateTime]::UtcNow.ToString('o');mode=$Mode;pid=$p.Id;cpu_seconds=[math]::Round($p.CPU,3);working_set_bytes=$p.WorkingSet64;private_bytes=$p.PrivateMemorySize64;system_cpu_load_percent=$load;runner_workers=$workers}
        Add-Content -LiteralPath $monitor -Value ($row|ConvertTo-Json -Compress)
    }
    Start-Sleep -Seconds 1
    $p.Refresh()
}
$p.WaitForExit()
$exit=$p.ExitCode
[ordered]@{mode=$Mode;pid=$p.Id;exit_code=$exit;report=(Test-Path -LiteralPath $report);stdout=$stdout;stderr=$stderr;monitor=$monitor}|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $OutDir "$Mode-execution.json")
exit $exit
