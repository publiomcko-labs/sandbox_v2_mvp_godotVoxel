# Operator-local window; never run as a runner job or elevate a runner service.
# This script does not change CI-OPT-1-R1, GPU service, labels or permissions.
param(
    [Parameter(Mandatory)][ValidateSet('Check','Enter','Exit')][string]$Mode,
    [switch]$DispatchSuspended
)
$ErrorActionPreference='Stop'
$repo='publiomcko-labs/sandbox_v2_mvp_godotVoxel'
if ($env:COMPUTERNAME -ne 'DESKTOP-SAFGO15') { throw 'wrong host' }
$names=@('DESKTOP-SAFGO15-cpu-01','DESKTOP-SAFGO15-cpu-02','DESKTOP-SAFGO15-cpu-03')
function Resolve-CpuServices {
    $all=@(Get-CimInstance Win32_Service)
    $found=@()
    foreach($n in $names) {
        $suffix=$n.Substring($n.Length-6)
        $matches=@($all | Where-Object {$_.PathName -like "*\sandbox-v3\$suffix\*" -and $_.PathName -match 'RunnerService\.exe'})
        if($matches.Count -ne 1){throw "CPU service ambiguity: $n"}
        $found+=$matches[0]
    }
    return $found
}
function Read-Runners {
    $v=gh api "repos/$repo/actions/runners?per_page=100" | ConvertFrom-Json
    if($LASTEXITCODE -ne 0){throw 'runner inventory unavailable'}
    $found=@($v.runners | Where-Object {$names -contains $_.name})
    if($found.Count -ne 3){throw 'runner inventory incomplete'}
    return $found
}
$services=Resolve-CpuServices
if($Mode -eq 'Enter'){
    if(-not $DispatchSuspended){throw 'operator must first suspend new dispatches and drain queued/running work'}
    $r=Read-Runners
    if(@($r | Where-Object {$_.busy -or $_.status -ne 'online'}).Count){throw 'CPU pool not idle/online; do not stop jobs'}
    $workers=@(Get-Process Runner.Worker -ErrorAction SilentlyContinue)
    if($workers.Count){throw 'worker running on host; wait for completion'}
    $pending=@(gh api "repos/$repo/actions/runs?status=queued&per_page=100" | ConvertFrom-Json)
    if($LASTEXITCODE -ne 0 -or $pending[0].total_count -ne 0){throw 'queued runs remain; no exclusive window'}
    # Explicit local administrative operation, after dispatch freeze and idle checks.
    foreach($s in $services){
        if(@(Read-Runners | Where-Object {$_.busy}).Count -or @(Get-Process Runner.Worker -ErrorAction SilentlyContinue).Count){throw 'new work detected; abort, no further stop'}
        Stop-Service -Name $s.Name -ErrorAction Stop
    }
}
if($Mode -eq 'Exit'){
    foreach($s in $services){Start-Service -Name $s.Name -ErrorAction Stop}
}
$services=Resolve-CpuServices
$r=Read-Runners
$workers=@(Get-Process Runner.Worker -ErrorAction SilentlyContinue).Count
$record=[ordered]@{utc=[DateTime]::UtcNow.ToString('o');host=$env:COMPUTERNAME;mode=$Mode;services=@($services|Select-Object Name,State);runners=@($r|Select-Object name,status,busy);workers=$workers}
$record|ConvertTo-Json -Depth 4
if($Mode -eq 'Enter' -and (@($services|Where-Object State -ne 'Stopped').Count -or $workers)){throw 'exclusive window not verified'}
if($Mode -eq 'Exit' -and @($services|Where-Object State -ne 'Running').Count){throw 'CPU service restart incomplete'}
